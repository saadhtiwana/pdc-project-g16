// A push to main starts this. A new score in live/now.txt becomes new advice, and nobody touches a key.
pipeline {
    agent any
    options {
        disableConcurrentBuilds(abortPrevious: true) // a newer score makes the old search useless
        timeout(time: 14, unit: 'MINUTES')
    }
    environment { IMAGE = "localhost:5000/doosra:${BUILD_NUMBER}" }
    stages {
        stage('Build') { steps { sh 'docker build -t $IMAGE .' } }
        // Wrong advice is worse than none, so a wrong answer stops everything here.
        stage('Test') { steps { sh 'docker run --rm $IMAGE python3 test_engine.py' } }
        stage('Search') {
            steps {
                sh '''
                    docker push -q $IMAGE
                    sed "s|IMAGE|$IMAGE|; s|NUMBER|$BUILD_NUMBER|" live/search.yaml | kubectl apply -f -
                    kubectl -n psl wait --for=condition=Succeeded --timeout=10m mpijob/search-$BUILD_NUMBER
                    kubectl -n psl logs job/search-$BUILD_NUMBER-launcher | grep '^{"group"' > advice.json
                '''
            }
        }
        stage('Show') {
            steps {
                sh '''
                    kubectl -n psl create configmap advice --from-file=advice.json --dry-run=client -o yaml | kubectl apply -f -
                    sed "s|IMAGE|$IMAGE|" live/page.yaml | kubectl apply -f -
                    kubectl -n psl rollout status deployment/captain --timeout=3m
                    kubectl -n psl delete mpijob -l "app=search,build!=$BUILD_NUMBER"
                '''
            }
        }
    }
    post {
        unsuccessful { sh 'kubectl -n psl delete mpijob search-$BUILD_NUMBER --ignore-not-found' }
        always { sh 'docker image prune -af --filter until=24h' }
    }
}
